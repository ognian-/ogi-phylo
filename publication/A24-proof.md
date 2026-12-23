# A24 · How much can we prove before solving another LP?

[Campaign](A24-B24.md) · [A23 ledger](A23-proof.md) · [Frozen second-order comparison](../tests/topology_family/a24_order_protocol.txt) · [Proof replay](../tests/topology_family/a24_proof.sh)

**We can often ask about a whole group of clades and then remove its expensive members by arithmetic alone.** On d10, after a common conditional pass, this left 0.399% of the candidates across 92 surviving parents. It used many cheap trials and no new LPs. This follow-up was motivated by the results of a frozen comparison. Its cost and its retrospective status matter.

## What survives an earlier proof?

Use 297 named tips, binary rooted trees with unordered children, a charged reference and target 628. An address fixes required clades $N$ and bans $B$. The same tree cannot appear in two surviving regions of this partition. Additional restrictions take the form of an indicator

$$
I_S = \sum_u c_u [N_u,B_u].
$$

A negative coefficient is an inclusion-exclusion term. The expression as a whole has values zero or one. Reconstruct the 2,873 addresses from [three A23 tables](A23-B23.md) and check the effective count of every signed region. The [concentration table](A24-B24/d10-concentration.tsv) counts 230 affected addresses with 56 distinct named predicates made up of 227 terms. The 96 heaviest addresses account for 76.48% of the effective upper. These figures correct the previous summary. The A23 total is unchanged.

To price a clade $x$ on $S$, compute

$$
w_x=\sum_u c_u\,\# [N_u\cup\{x\},B_u].
$$

The [local calculation](../tests/topology_family/a24_volume.py) works on one multifurcation of each term. A new clade crossing a required clade has count zero. A displayed clade has full count. Otherwise write the clade as a set $X$ of immediate children of its least required ancestor. Replace just that ancestor's factor by a product of two factors, one over $X$ and one over the remaining children plus the contracted $X$. A contained ban goes inside. A disjoint ban stays outside. A containing ban moves outside with $X$ replaced by one child. A crossing ban holds automatically. A ban on $X$ itself makes the event impossible. If the original term is empty, the restricted count is zero without a division.

This reuses the [two exact local recurrences](../tests/topology_family/a23_bans.cpp). They agree with 12,288 small hierarchy substitutions. A [literal check](../tests/topology_family/a24_guards.py) enumerated 945 rooted trees on six tips and checked 287 signed covers, 271,215 membership values and 16,072 conditional marginals. The existing disjunction audit adds 14,336 prefix checks.

## One comparison fixed before the second answers

Start with the 96 heaviest addresses, keeping closures. Order site clades by increasing $w_x$, breaking ties by mask. Use the [24-query disjunction search](../tests/topology_family/a24_search.py) and keep every untested first member of the last licensed disjunction. This common pass cost 1,453 trials including 1,323 LPs and 90,325 simplex pivots. It reduced the panel from 1.202481 × 10⁵³³ to 3.356820 × 10⁵²⁹, a factor of 3,582.20. Four parents closed. The 558 surviving physical pieces reproduce the same count as the compressed signed expression.

For each remaining parent with effective language $S$, hold out the active pivots from this first disjunction. Use half the remaining menu rounded up. Any batch $D$ gives a licensed reduction if omitting all of it is proved impossible. A failed trial preserves every tree. Its **potential** reduction is known beforehand,

$$
L(D)=\#\{T\in S:T\text{ displays no member of }D\}.
$$

In the [locked experiment](../tests/topology_family/a24_portfolio.py) use the original order, a new order conditioned on $S$, a historical frequency ranking, and a deterministic shuffle. Frequency counts membership in earlier proved disjunctions contained in the remaining menu. The selector maximizes $L(D)(1+h(D))$, where $h$ counts earlier proved disjunctions entirely covered by the prefix. Same-box precedents have weight five, the rest weight one. Take the final proved omission per A23 address and trial file. The [seal](A24-B24/d10-orders.sha256) covers the menu, compressed survivors, initial order and trials, protocol and code. Earlier successes are predictors only. A24 checks every multiplier and every pressure decision at the recipient.

| Second order | Trials | Strict | Reduced parents | Sequential pivots | Surviving upper |
|---|---:|---:|---:|---:|---:|
| Original | 92 | 57 | 57 | 2,315 | 2.262246 × 10⁵²⁹ |
| Conditional | 92 | 57 | 57 | 19,069 | 2.459469 × 10⁵²⁹ |
| Historical frequency | 92 | 92 | 83 | 0 | 1.987888 × 10⁵²⁹ |
| Shuffle | 92 | 92 | 83 | 2,897 | 1.749811 × 10⁵²⁹ |
| Predicted choice | 92 | 87 | 87 | 4,877 | 1.795431 × 10⁵²⁹ |
| Best single in hindsight | 92 | 87 | 87 | 14,057 | 1.101980 × 10⁵²⁹ |
| Intersection of the four | 368 | 298 | 87 | 24,281 | 1.081421 × 10⁵²⁹ |

[Totals](A24-B24/d10-policy.tsv) · [Per parent](A24-B24/d10-by-root.tsv) · [Contrasts](A24-B24/d10-contrasts.tsv)

The predicted arm beat frequency on 35 parents and tied the other 57. Against shuffle it won 45, tied ten and lost 37. The aggregate favored shuffle. Omitting each box in turn gave the prediction an advantage over shuffle in only two of eight comparisons. The prediction improved on each unshuffled control in all eight. One shuffle is insufficient to infer a general advantage for randomization.

The arms share a warm basis. Of the 368 billed trials, 339 distinct address and omission pairs occurred. All duplicates agree on strictness. Sequential pivots show actual work in this stream and depend on arm order. Predictions require additional counts and historical matching. The single-arm rows reconstruct distinct decisions from this shared run. No independent wall-time ordering follows.

## An arithmetic shortcut revealed by the controls

Every historical frequency trial closed by the [existing A19 pressure test](../tests/topology_family/a19_repack.py) alone. This screen removes incompatible projected options, charges unavoidable unary and block debits, and propagates clades shared by every still-affordable option until nothing changes or it obtains a contradiction. A deficit below zero or incompatible forced clades licenses an exclusion.

Two [exploratory controls](../tests/topology_family/a24_gate.py) reuse the measured panel.

* Screen the four offers per parent and take the largest directly proved reduction. This leaves 1.771900 × 10⁵²⁹. Allow one further solve only where some unpriced offer can do better and choose the largest potential reduction. The 85 additional LP calls leave 1.317331 × 10⁵²⁹. This comparison uses outcomes of the existing trials.
* Begin with the historical frequency offer. Try removing one clade at a time in decreasing conditional mass. Keep a removal only when the smaller disjunction has its own arithmetic proof. This uses 3,570 tests including the starting screen, plus 92 final rechecks. It leaves 283 members across all 92 groups and **1.339383 × 10⁵²⁷ candidates**. Large groups were doing well at forcing contradictions while retaining unnecessarily expensive members.

The [trim ledger](A24-B24/d10-gate.tsv) is post hoc. The global assembly takes the smaller of the fully priced intersection and the trimmed cover on each parent. This improves 49 parents over the portfolio and leaves 1.283010 × 10⁵²⁷. The 84.29× gain over the portfolio uses extra work. There is no assumption of independence and no subtraction of intersecting gains.

## Reaching the remaining addresses

The following passes keep the 96 original parents out of their queues.

1. For the next 384 heaviest regions and 32 further regions with the largest chart estimates, [offer as many cheap pivots as possible](../tests/topology_family/a24_threshold.py) with summed conditional marginal at most one thousandth of the effective volume. On failure allow a tenth. A successful omission proves that the true survivor count is at most that sum by the union bound. The signed difference gives the tighter exact count of this restricted language. 352 passed the first budget and 64 the second. These 480 trials reduced their aggregate 130.03×.
2. On the [next 512 addresses](../tests/topology_family/a24_transfer.py) use a budget of one hundredth and no new optimizer call. Of these, 110 closed the omission by pressure. Reuse up to three dual proposals from the first outer slice ordered by twice the symmetric difference in positive signs plus the symmetric difference in negative signs. Drop newly trivial rows, recompute every right-hand side, capacity and integer denominator, then verify the packing. The [transferred prices](A24-B24/d10-duals.tsv) proved 258 further disjunctions, leaving 144 unchanged. This cut the panel by 3.42×. An omission proof keeps the trees displaying at least one member. It does not eliminate an entire address.
3. [Recompute all effective priorities](../tests/topology_family/a24_residual.py) and repeat the two conditional budgets on 256 regions. This improved 248 addresses by an aggregate factor of 9.93 over the panel.
4. Test [arithmetic trimming](../tests/topology_family/a24_pressure.py) across **all 2,777 nonpanel addresses**. For scheduling only, rank by the marginal among physical resolutions with the original required clades and no bans. Start with all compatible candidates. Try discarding whole intervals, visiting the more expensive half first on failure. The proof always restores the actual bans. Each final disjunction was independently retested at its original address. The [screen ledger](A24-B24/d10-pressure.tsv) groups the result by final width. It took 84,573 screen calls including final rechecks to reduce 212,076 offered clades to 8,731. Only 215 regions had a singleton. The others demonstrate why it is useful to retain disjunctions as first-class restrictions.

The [work table](A24-B24/d10-work.tsv) records the priced passes. The transfer and arithmetic-only work is additional. The broad arithmetic scan was an extension after seeing the common panel's performance.

## Global accounting and replay

[Assembly](../tests/topology_family/a24_assemble.py) keeps each address in its original physical scope. When every positive term of a nonempty indicator requires a sign, promote that sign to the explicit address. A tree whose indicator is one must satisfy some positive term. Intersect the whole expression with the promoted signs, check equal volume, and discard the extra predicate only if the resulting physical region has equal volume. The assembly checks every final explicit count independently and recomputes every signed restriction. It applies [integer and LP exclusions](A24-forecast.md) at the A23 leaf and [higher-order exclusions](A24-modes.md) at the older wave-14 ancestor. Only surviving descendants can be removed.

The broad arithmetic scan alone reduced the remaining upper 8.70×. The 204 proved A23 exclusions removed 200 further live addresses and the four older quartet exclusions removed two more. At that point 16 addresses held 86.18% of the remaining 5.879521 × 10⁵²⁸, with 41.84% in a single address. We therefore [recomputed the signed clade prices](../tests/topology_family/a24_refresh.py) on those 16 and ran the same 24-query search once more. This exploratory pass made 242 trials with 112 strict answers and 16,725 pivots. It improved [all 16 addresses](A24-B24/d10-refresh.tsv), reducing their combined upper 38.01×. The [final recount](../tests/topology_family/a24_finish.py) intersects the new cover with each old predicate, verifies all replacements, and retains the other expressions intact.

The resulting upper is **9.459883 × 10⁵²⁷**, a 6.22× reduction in this last step and **166,212×** over A23. The 2,667 surviving addresses still span all 16 boxes. Of these addresses, 2,660 require signed filters with 7,723 terms in total. Counting the explicit signs alone gives 5.520320 × 10⁵³⁶. The largest address now holds 12.39% of the effective upper and the largest 96 hold 78.58%. Boxes 43 and 46 together account for 74.02%.

Keep **leaves-16.tsv, origins-16.tsv and filters.tsv** together. The origin and child identify the two pricing scopes. The filter column identifies a signed predicate by box, piece and path. A dash means no extra restriction. The [stages](A24-B24/d10-frontier.tsv), [by-box counts](A24-B24/d10-boxes.tsv) and [concentration](A24-B24/d10-concentration.tsv) refer to candidate upper bounds at 628. They establish neither that 628 is realizable nor that every surviving topology achieves it.

Run [the proof driver](../tests/topology_family/a24_proof.sh) after regenerating the forecast and modes directories as in the [campaign replay](benchmark-a24-b24.sh). The default replay checks numerical receipts with integer arithmetic. The optional refit requires the same SciPy solver and can change a basis and the subsequent receipt sequence. Archive checking verifies pinned inputs and derived ledgers. Reconstructing the full proof additionally requires replaying the parent campaigns.
