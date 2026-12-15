# Neutral contacts on the archived donor grammars

**Protect the positive prefix when seats are scarce.** An eight-contact panel around the strongest interaction partner recovered the four-contact 59,412 Startmat tree. Keeping two seats for contacts with zero immediate gain changed nothing on that menu. On the smaller FH menu it displaced exactly the voter needed to save a point. These fixed donor experiments test one proposal and verification step. They establish feasible upper scores on the original observations.

[Driver](wait_frozen.py) · [Frozen commands and input digests](../../../ogi-phylo-results/atg-wait.5ey9ExxY/frozen/PLAN.json) · [All 72 calls](../../../ogi-phylo-results/atg-wait.5ey9ExxY/frozen/runs.tsv) · [Offline opportunities](../../../ogi-phylo-results/atg-wait.5ey9ExxY/frozen/opportunities.tsv)

## Protocol

We reused the [rank study](rank_frozen.md) source and donor bytes in the original order. F is the 59,416 literal, H the graft DAG and B the portfolio literal. FBH reverses the two FHB donors, so the two orders supply a consistency check on one pool. The other cases include two stronger Startmat combinations, all ten d-series cases and two additional d4 orientations. The [archived wide control](../../../ogi-phylo-results/atg-route.tAtovJ2i/frozen/controls.tsv) allowed 47 additional contacts. Ordinary repair and exchange tied that control on score in all 18 cases.

Each process kept the best exact degree-two result. It chose the [positive-interaction partner](rank_frozen.md) and priced every choice of up to three panel contacts with or without this partner in the grammar. The positive arm uses up to eight largest positive conditional gains. Slots reserves up to two places for different slots with zero immediate gain, favoring the same parent as the partner. Random reserves the same number, choosing by seeded hash without regard to slot. Each of those three arms had independent triple trials disabled. Slots4 also tried up to four triples with disjoint slots and flat pairs, prioritizing a common parent. All arms used seed 799403361, 5 billion work units, 4 GiB and 180 seconds per call.

## Scores

| Menu | Contacts | Unmarked | Degree two | Positive | Slots | Random | Slots4 | Wide |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| FHB or FBH | 18,377 | 59,416 | 59,414 | 59,412 | 59,412 | 59,412 | 59,412 | 59,412 |
| FH | 13,734 | 59,416 | 59,415 | 59,414 | 59,415 | 59,415 | 59,415 | 59,414 |
| FB | 1,706 | 59,416 | 59,414 | 59,414 | 59,414 | 59,414 | 59,414 | 59,414 |
| Startmat | 2,824 | 59,407 | 59,407 | 59,407 | 59,407 | 59,407 | 59,407 | 59,407 |
| Cross | 17,460 | 59,406 | 59,406 | 59,406 | 59,406 | 59,406 | 59,406 | 59,406 |

All 72 calls completed and produced natively verified trees. Positive tied wide 18 times. Each other arm tied 17 times and lost one point on FH. The panels improved on degree two in both FHB orders with every arm and on FH with positive only. None of the 60 independent triple trials improved the score.

Every Startmat score includes one unit on the reference edge. The twelve d-series menus and the last two Startmat menus had no partner with a positive vote. These runs give checks on cost and safe fallback, with very little separation among selectors.

On FHB, partner 10572 had six positive voters. The first five already include 3371, 8117 and 12271, which suffice for 59,412. A [separate Python reconstruction](../../../ogi-phylo-results/atg-wait.5ey9ExxY/frozen/audit.log) using `root_qualify.verify_witness` on [the slots witness](../../../ogi-phylo-results/atg-wait.5ey9ExxY/frozen/FHB/slots/run/witness.pb) recovered root 13, those three contacts plus 10572, the original named observations, the same total and reference cost one. This tree differs bytewise from the archived wide witness.

For a fixed optional partner, call a set of up to three other contacts minimal if dropping any member strictly worsens its price. Of 123 nonempty minimal sets on FHB, 97 contain a contact with zero immediate gain. The best such set scores 59,413. The unconditioned frontier also has 68 improving triples with flat pairs. The four independent trials all began with contacts 377 and 380 and none improved on 59,416. Local concentration can spend every trial on one unproductive prefix. A useful next control would deliberately vary the first two slots between trials.

On FH the ordered voters were 6042, 6183, 7857, 7858, 7859, 7860 and 13705. All had equal individual gain. With partner 7898 the first six top out at 59,415. Voters 6042 and 13705 together reach 59,414. There are nine minimal sets here and none uses a neutral contact. Filling spare seats after retaining all positive voters would preserve this gain at the same panel size. This conclusion is retrospective. The results on deliberately hidden interactions need separate consideration.

## Work

The FHB base grammar and chart used 129,882,717 and 97,870,585 units. Selection and repricing are incremental on that chart. The final column includes loading, base repair, discovery, publication and verification.

| FHB arm | Select | Price panel | Independent triples | Total work |
|---|---:|---:|---:|---:|
| Positive | 5,263 | 8,941,759 | 0 | 1,623,024,573 |
| Slots | 922,457 | 9,177,719 | 0 | 1,624,177,727 |
| Random | 922,457 | 9,191,697 | 0 | 1,624,191,705 |
| Slots4 | 922,457 | 9,177,719 | 5,684,046 | 1,629,861,793 |

FHB slots consumed 4.5% fewer charged units than archived wide at 1,700,466,586. Incremental discovery consumed only 0.62% of the slots call. The wide comparison includes different code paths for proposing and writing a tree. On FH the positive arm spent 5,320,995 units on discovery versus 4,182,900 for slots, yet its complete call also cost less because the winning tree changed. CPU and elapsed seconds in the archive are descriptive under concurrent host load.

Across all 18 menus positive used 9,364,633,818 units against 9,527,221,136 for wide. Slots used 9,375,694,102. Adding independent probes raised slots work by 26,253,365. The maximum native allocation reported was 265,401,376 bytes. The two FHB orders account for most of the apparent aggregate saving against wide, so the 1.7% difference for positive should not be extrapolated to other menus.

## Reproduction

The [evidence manifest](../../../ogi-phylo-results/atg-wait.5ey9ExxY/frozen/SHA256SUMS) covers logs, timings, reports, traces and witnesses. The capture plan pins the primary executable, source and donor bytes, earlier tables and capture script. The executable predates a change that charges the flat parent scan one member at a time. This change preserves completed work counts. The grader checks every trace against native verification, the earlier catalog, partner, degree-two optimum and wide control. It reprices the panel, selected contacts and trial triples against the archived subset frontier on 17 menus. Cross has no comparable independent frontier. The optional physical audit rebuilds the FHB union and checks its published slots tree.

```sh
Q=../ogi-phylo-results/atg-wait.5ey9ExxY
python3 -B docs/atg/wait_frozen.py grade "$Q/frozen"
python3 -B docs/atg/wait_frozen.py audit "$Q/frozen"
python3 -B docs/atg/wait_frozen.py capture /tmp/new-frozen --binary "$Q/primary/install/bin/larch3" --cpus 10,12
python3 -B docs/atg/wait_frozen.py grade /tmp/new-frozen
```
