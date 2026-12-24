# B30 · When may an exact reply survive a grant?

**On ambiguous menus, test the physical vectors for a common scale before choosing replies again.** The test cut median local CPU time by 41% and 57% on the two B30 panels while retaining all numeric prices and every named optimum. Use direct pricing and selection for historical and unpaid menus after bulk changes. Copying results across old equal-price classes without checking would have mispriced 73 contacts.

## Menus and changes

The [protocol](../tests/topology_family/b30_reply_protocol.txt) uses B29 for development and B30 for the new histories. Work within one [verified accepting chart](A30-B30/b30-reply-build.tsv) per comparison. Disable all new named splits to recover the inherited grammar. A grant activates every physical placement of a split. The B30 chart has 415,581 states and 30,924,097 products, including 919,633 products enabled by the 918,723 grants. Counts are of named trees at score 629 within the grammar. Price reuse requires the same states, placements and menu identities. Rebuild on a different chart.

The [native replay](../tests/topology_family/b30_reply.cpp) starts with the first intact double of the first adaptive stream, the full union and the common base, each from the inherited grammar. B29 adds P0 and Y0 separately to the base. B30 adds the common 400,000-attempt prefix of each pair to the base, then branches to the complementary C and adaptive Y endpoints. Repeat with all four prefixes pooled, then both pooled extensions. These are five development and eighteen [new updates](A30-B30/b30-reply-flow.tsv). All sixteen shared B30 base, prefix and extension endpoints match the separate acquisition counts. The full union also matches the native inside and outside values of every state. The branches overlap.

The [four panels](A30-B30/b30-reply-menus.tsv) cover different decisions.

- Historical reopens both original leads of the first 773 prior balanced cases. Only the tested rights are withheld.
- Ambiguous selects up to six lower and six upper splits with priority for distinct supports as in [B29](B29-replies.md). Keep all placements, including those with zero current mass. B30 starts with 6,100 positive contacts out of 6,474 at 243 middles, with 517 cases and 17,808 legal paths.
- The [additional menus](../tests/topology_family/b30_reply_markets.hpp) (`heldout`) remove those selected splits at the same middle. Take up to eight remaining per side in reverse literal order and require at least two on each side. That leaves 75 middles with 4,131 positive contacts out of 4,379, 168 cases and 15,610 paths. Four menus have no positive cell. Both ambiguous panels freeze these split lists at the inherited projection.
- Unpaid uses observed intact doubles when both rights are still absent. A middle needs two or more offers. B30 reproduces 5,077 tied crosses, 5,506 lead pairs at 2,148 middles, 526 balanced purchases and 1,709 paths. Both leads shared a best reply in 265 cases. Joint pricing beat the first direct path in 34.

The extra panel tests different choices at the same middle. There is substantial [overlap across charts](A30-B30/b30-reply-controls.tsv). Of 2,527 B30 main split occurrences, 2,524 were in the corresponding B29 panel. Of 1,144 extra occurrences, 1,083 were B29 extras and two were in the B29 main panel. The fresh histories test generalization to new updates. This is limited evidence about unseen middle structures.

## The scale test

At a given middle, let $L_l$ collect the products of child inside counts for each placement of lower split $l$. Let $U_u$ collect the parent outside times sibling inside for upper split $u$. Both vectors are indexed by physical state. Use the remaining inside and outside vectors $I,O$ after withholding, or zero for the two ambiguous panels. A contact has price $H(l,u)=L_l\cdot U_u$ and a purchase has value $V(l,u)=H(l,u)+L_l\cdot O+I\cdot U_u$. For two disjoint purchases add both values and both crossed contacts.

The [certificate](../tests/topology_family/b30_reply_engine.hpp) requires the same active names. Check explicit offers for equality on historical and unpaid menus. At every physical state $s$, preserve zeros. Require one positive ratio $\alpha_s$ from prior to current for all nonzero lower entries including $I_s$, and one $\beta_s$ on the upper side including $O_s$. Require $\alpha_s\beta_s$ to be the same across all states with both sides nonzero. Use integer cross products. A state missing one side contributes zero to all relevant dots. Require a contributing state for success.

Every term of every dot then acquires the same positive factor. This preserves $H$, the singles, $V$ and the joint values up to that factor. In the ambiguous panels this also proves the same positive offers. All local orders, ties and complete winning sets survive. Factors can differ between middles, so **redo global ordering and reservation**. The test is sufficient. Moving mass between states can also preserve a dot. The four empty menus per update fall back to an exact table check.

Six methods return the same complete numeric and named outputs.

| Method | Pricing and selection |
|---|---|
| Direct | Price every enabled cell, sort and decide afresh. |
| Post | Price directly, then reuse a decision for an identical or uniformly scaled pair of tables $H,V$. |
| Current | Merge equal current vectors on each side for pricing only. Use Post for decisions. |
| Prior | Try the saved equal-vector representative only if still enabled and exactly equal now. Otherwise recompute. Use Post for decisions. |
| Proof | Apply the state test and still calculate all prices directly. Fall back to Post when the test fails. |
| Factor | Apply Proof. On identity copy prices. On scale, zero stays zero. Compute one current dot per distinct positive old $H$ and copy within its class. On failure compute all prices. |

## Stale prices and decisions

Across the 17 bulk changes **all 386,088 positive retained contacts changed**. These are observations over overlapping updates. The [old-class control](A30-B30/b30-reply-equalities.tsv) groups surviving contacts by old $H$ at each middle and uses the first survivor's fresh value. Of 210,575 such copies, 73 would be wrong. In one [ambiguous example](A30-B30/b30-reply-examples.tsv), cells 12 and 24 started with equal prices. At the union, cell 24 was worth exactly $229/228$ times cell 12.

| B30 bulk panel | Cells | Positive | Incorrect old-class copies | Dots with Current | Dots with Factor | State proofs |
|---|---:|---:|---:|---:|---:|---:|
| Historical | 133,603 | 133,603 | 8 | 72,850 | 132,058 | 287 |
| Ambiguous | 110,058 | 103,700 | 39 | 48,755 | 64,250 | 2,178 |
| Extra | 74,443 | 70,227 | 24 | 19,658 | 33,748 | 799 |
| Unpaid | 78,558 | 78,558 | 2 | 62,784 | 77,517 | 1,125 |

The [method ledger](A30-B30/b30-reply-methods.tsv) counts every enabled cell once as a dot, copy, proved zero or identity. Prior rejected 423 saved representatives, including 409 no longer enabled on unpaid menus. Reusing an old equality without checking current inputs is unsafe even on a fixed menu.

On the union alone all 18,090 positive fixed-panel contacts changed and unchecked copies would misprice 27. The [transfer ledger](A30-B30/b30-reply-transfer.tsv) counts changes once per middle and update for unchanged menus. On the main ambiguous panel, union growth changed ten lead tie sets, seventeen joint winner sets and fifteen ordered choices. Five stale choices lost strictly. On the extra panel these counts were one, two, two and one. Over all bulk branches there were 30 strict losses on the main panel and three on the extra panel. A strict loss requires the same lead pair and a legal old choice below the current best. Separately, unpaid menus changed 17,367 times and the reserved set gained or lost 5,669 members over the bulk updates.

## Local cost and total work

Each of the six methods runs once in each position over six rounds per branch and panel. [Paired thread CPU times](../../ogi-phylo-results/larch3-A30-B30.H0IyfLus/replies/reply-timing.tsv) include rebuilding active menus and physical weights, checking the shortcut, producing numeric prices, decisions and reservations, and releasing the result. They assume the chart, slot lists, previous answer and new counts are ready. They exclude the common count pass, audits and output. Charge each [saved index](A30-B30/b30-reply-prepare.tsv) once per parent, split over its actual children. The B30 initial state has three children, the base five, and each individual or pooled prefix two. The ledger also gives free and full setup charges. Storage estimates include the vector arrays and their capacities, excluding allocator and construction overhead.

The [cost summary](../../ogi-phylo-results/larch3-A30-B30.H0IyfLus/replies/reply-costs.tsv) takes the median of paired ratios within each update, then the median over updates. Below one favors the tested method. Exclude the empty unpaid union. These are measurements on a busy shared host.

| Bulk panel | B29 Proof / Direct | B30 Direct ms | B30 Post / Direct | Current / Direct | Prior / Direct | Proof / Direct | Factor / Direct |
|---|---:|---:|---:|---:|---:|---:|---:|
| Historical | 1.143 | 15.39 | 1.121 | 1.143 | 1.149 | 1.164 | 1.209 |
| Ambiguous | 0.662 | 17.05 | 0.654 | 0.644 | 0.650 | 0.592 | 0.607 |
| Extra | 0.528 | 11.56 | 0.516 | 0.508 | 0.507 | 0.429 | 0.448 |
| Unpaid | 1.078 | 21.63 | 1.038 | 1.051 | 1.082 | 1.085 | 1.123 |

**Proof was faster than Direct in all 204 paired B30 bulk trials on ambiguous menus.** It also beat Post in the median paired comparison on each of the 34 panel updates, with ratios 0.907 and 0.830 across updates. It saved the cost of checking thousands of integer price ratios. On the main panel the state test reduced the remaining checks from 125,082 to 8,088 over all bulk changes. Historical and unpaid menus have many fewer reusable decisions per test.

A separate [exploratory control](../tests/topology_family/b30_reply_joint.txt) fixes the same state proof and varies only the numeric pricing. Use [linear search](A30-B30/b30-reply-linear.tsv) for old equal-price classes on the small rectangles of at most 64 cells and require exactly the same representatives as the ordered index. The [native comparison](../tests/topology_family/b30_reply_joint.hpp) rotates four methods over eight rounds per update. In the [matched results](../../ogi-phylo-results/larch3-A30-B30.H0IyfLus/replies/reply-joint-timing.tsv), ratios to Proof were 1.001 and 0.982 for Current on the main and extra panels, 1.008 and 0.986 for Prior, and 1.010 and 1.029 for Factor. With setup free, Factor reached 0.984 and 0.977. With full setup it cost 1.046 and 1.087. Current on the extra panel won 112 of 136 pairs, a small improvement worth testing on denser menus. The decision test accounts for most of the benefit.

For one intact double the [difference scan](A30-B30/b30-reply-work.tsv) again paid. It changed 24,966 inside and 98,030 outside values and agreed with every entry and changed-state mask from a full pass. The [count clocks](../../ogi-phylo-results/larch3-A30-B30.H0IyfLus/replies/B30/time.tsv) give 1.14 versus 6.84 CPU seconds for counting alone. All four local panels favored Proof in this single comparison. The bulk updates each changed over 403,000 outside values. The shared full passes took a median 6.63 CPU seconds, and initial chart, projection and menu setup took 26.59 seconds once. The ambiguous decision saving is measured in milliseconds.

## Verification and replay

The [audit](../tests/topology_family/b30_reply_audit.hpp) checks every trial against a separate [B29 evaluator](../tests/topology_family/b29_reply_prices.hpp), including physical masses, dots, offers, full lead ties, legal replies, every per-lead and joint optimum, ordered choices and reservations. The [path check](../tests/topology_family/b29_reply_audit.hpp) expands each joint purchase from the vectors. Three full native passes matched on the common deterministic ledgers. The second added the exploratory paired control and supplies the reported timings. A [fresh driver replay](../../ogi-phylo-results/larch3-A30-B30.H0IyfLus/replies/replicated/reply-costs.tsv) reproduced all twelve deterministic tables. Its B30 bulk Proof ratios were 0.589 and 0.428, again with all 204 pairs faster. Current with the same proof scored 0.995 and 0.974 relative to Proof.

The [read-only verifier](../tests/topology_family/b30_reply_verify.py) validates the [source and detailed output digests](A30-B30/b30-reply-sources.tsv), reconstructs grants and outstanding offers, reconciles the native purchases, reconstructs winning sets, checks work totals and paired trial schedules, and [reprices 43 development and 126 test examples](../tests/topology_family/b30_reply_control.py) using Python integers and rational ratios. Negative controls include changed support, inconsistent factors, corrupt prices and certificates, a damaged winner and a wrong strict-loss count. The native run also rebuilds the count and price tables. Both paths compare the twelve deterministic tables byte for byte.

From this checkout use Bash, C++20 with GMP and Python 3.11 or later with its standard library. The deterministic byte counts assume the same 64-bit C++ vector layout and capacity policy as the acquisition. The [driver](../tests/topology_family/b30_reply.sh) needs the saved B28 and B29 inputs and a completed B30 `enrichment` beside the output. Use a new or empty directory for native replay.

~~~bash
root=../ogi-phylo-results
run=$root/larch3-A30-B30.H0IyfLus
tests/topology_family/b30_reply.sh --check "$run/replies" "$root"
tests/topology_family/b30_reply.sh "$run/replies-replay" "$root"
~~~
