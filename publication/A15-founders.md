# A15 · d10 founders, delayed choices and coherent exchanges

[Experiment driver](../tests/topology_family/a15_founders.sh) · [Raw runs](../../ogi-phylo-results/larch3-A15-B15.PsYgo0iE/founder/) · [Archive checksums](A15-B15/d10-founder.sha256) · [A14 reference](A14-exchange.md)

**A constructive grammar now contains 4.978072476 × 10¹⁰⁰ distinct named trees scoring 629.** The count is exact for this grammar. The unrestricted score interval remains **628–629**. Until 628 is excluded, the number of global optima could be much smaller.

## New trees from production exchanges

| Input to the restricted search | Profile joins | Minimum | Named minimizers |
|---|---:|---:|---:|
| Seven original 629 founders | 1,458 | 629 | 2.756149 × 10²⁷ |
| Add individually neutral rooted nearest-neighbor interchanges (NNIs) | 12,281 | 629 | 4.183210 × 10⁷⁰ |
| Allow every NNI on the seven founders | 190,693 | 629 | 5.349086 × 10⁷⁰ |
| Allow every NNI on all 105 starts | 836,835 | 629 | 7.535146 × 10⁷⁰ |
| Recombine around every live parent–child contact once more | 7,815,475 | 629 | 5.124400 × 10⁹⁴ |

The [first chart](../tests/topology_family/a15_founder_grammar.py) pools unordered splits only at identical named clades. Each of the 590 NNIs per binary tree adds its new sibling pair and the parent split joining that pair to the third subtree. The union permits many simultaneous edits. Strictly increasing child-to-parent tip sets guarantee acyclicity. A tree has unique child clades and a unique response at each clade, so products of child counts and sums over distinct splits count topologies once. For each whole Fitch mask vector keep the minimum internal cost and sum all multiplicities at that cost. An identical vector at a higher price cannot contribute to a minimum. This accounts for the change in join count from the historical histogram, which retained every cost. Check one witness per solved chart by independent Sankoff with the literal reference.

**Keeping individually costly proposals matters.** Across seven founders, adding their worsening NNIs increases the count by 27.9% over pooling only neutral NNIs. A verified 629 tree uses eight splits absent from the neutral pool. In the 105 [separate single-start charts](A15-B15/d10-founder-grammar.tsv), pooling only neutral or worsening NNIs never beat the respective starting score. Pooling every NNI reached 629 in 42 cases including seven anchors. These observations distinguish the value of donor diversity from evidence for a strict two-edit gain.

The [second chart](../tests/topology_family/a15_founder_expand.py) keeps backpointers for every tie. At a fixed clade take one cheapest row. For any costlier row count sites where its mask has at least one base absent from the cheaper mask. That count bounds its possible stem advantage for every exterior assignment. Drop the costlier row only for a strictly larger internal cost gap. This reproduces the unfiltered seven-founder and 105-start counts in 142,536 and 434,885 joins. It then traces accepting productions from the reference. Each parent split and child split on the **same live state** supplies a coherent contact. Reopen both NNIs per contact. The 11,045 distinct contacts add 27,033 splits. One full [expansion](A15-B15/d10-founder-expansion.tsv) yields 11,337 live states, 78,821 productions and the final row above. The next 230,546 additions exceeded a 2.5 million join allowance. No optimum or count is claimed for that full pool.

### A smaller test avoids the oversized next chart

The [splice pass](../tests/topology_family/a15_founder_splice.py) starts from the first expansion's accepted grammar. At a live production joining `(X,Y)` to `S` try `((X,S),Y)` and its counterpart. Keep an alternative if the reconstructed parent has **identical internal cost and complete Fitch response**. This makes the replacement safe in every accepting exterior. Intern new children by named mask, full profile and cost. Freeze the original nominations, merge tied rules, then recount in increasing clade order. Multiple individually safe exchanges may coexist.

Of 2,548,594 state-specific tests, 445,588 preserve the parent response. The [result](A15-B15/d10-founder-splice.tsv) uses 34,722 states and 295,410 productions. Re-reading the [serialized DAG](../../ogi-phylo-results/larch3-A15-B15.PsYgo0iE/founder/expanded/splice.tsv) checks every split, disjoint tip coverage, child order, response, rooted price and integer count. One Sankoff-verified tree uses **80 new productions**. The resulting sublanguage has just over 970,000 times as many 629 trees as its input. It makes no claim to cover the full second expansion.

## Matched starts and independent native controls

The [A4 replay](A15-B15/d10-founder-a4.tsv) reproduces the original 82 runs through the pinned A14 optimizer, including every start and witness hash and both work columns. The ten [paid TBR histories](strassen-founders.md) reproduce all 69 exhaustive scans, including the terminal no-gain scans, all hashes and 77,560,761 work units. Four selected moves changed both ends. With eight new shuffle seeds, 6/13 warm released starts displaying box 42 recovered 629, versus 5/19 elsewhere or unmatched. The original comparison was 7/16 in each group. Neither cold panel recovered 629. Duplicate starts and shared shuffles preclude independent-trial claims.

[Generate](../tests/topology_family/a15_founder_starts.py) 105 unique trees from the seven paid 629 endpoints. The 84 matched starts use two replicates per radius and founder, each with a common linked NNI pair followed by controlled one- or nine-unit displacements. Match initial score and number of displaced clades within triples. The 640 arm retaining all eight priorities uses an alternative nine-unit displacement. The other two share the loss of the same priority. Also retain seven unchanged anchors and construct 14 distant starts by imposing box 12 or 22. These last two groups are stress tests. No search enforces any box.

| Matched starts | Count | Native single-founder hits | Exhaustive TBR hits | Median single work to 629 | Median TBR work to 629 |
|---|---:|---:|---:|---:|---:|
| 631 · box 42, all eight | 14 | 14 | 14 | 1,865,234 | 2,211,289 |
| 631 · box 42, seven | 14 | 14 | 14 | 1,904,213 | 2,172,882 |
| 631 · box 37, eight | 14 | 14 | 14 | 1,854,336 | 2,178,328 |
| 640 · box 42, all eight | 14 | 14 | 14 | 2,340,997 | 3,271,682 |
| 640 · box 42, seven | 14 | 14 | 14 | 2,055,603 | 3,283,125 |
| 640 · box 38, seven | 14 | 14 | 14 | 1,956,720 | 3,283,758 |
| 643 · box 22 | 7 | 2 | 7 | 5,092,168 | 4,304,823 |
| 644 · box 12 | 7 | 0 | 7 | — | 1,103,745 |

The [native results](A15-B15/d10-founder-native.tsv) record first recovery among successful runs, rounded here to whole producer work units, plus full charges. The two work meters differ. On the shared machine, median first-hit native elapsed times across each matched group ranged from 74 to 98 ms for summed single-founder events and 131 to 202 ms for cumulative TBR scans. Timings are descriptive. The full runs charge 356,320,034 single-founder units including audit and 387,786,071 TBR units over 348 scans. All fresh TBR searches recovered 629, with no selected two-ended move. The independent physical audit repriced 1,015 distinct files, including intermediate verified founders. Distant starts were constructed by moving clades and can have simple reverse moves. Their recovery alone does not establish a general advantage.

## What order reveals

The [bounded experiment](../tests/topology_family/a15_founder_orders.py) scores all 590 root-preserving NNIs. Use up to six improving proposals, six nearby neutral, four further neutral and enough nearby costly proposals to fill 18 places. Add six dormant actions named by new clades in single edits, without their future prices. Every action specifies exact cut and graft masks. Both must still exist, be disjoint and give a nontrivial regraft. Rebuild the affected paths and charge the reference. Consume each action at most once. Enumerate **every** legal order to depth three including stop at every depth. Each path permits up to three successful edits, with illegal actions excluded. The scan ledger charges all failed probes separately.

Among [4,725 unordered neutral pairs](A15-B15/d10-founder-orders.tsv), 78 failed in both orders, 251 worked in one, 4,050 commuted and 346 reached different trees. Of the latter, 253 changed which third edits were legal, seven changed the immediate price and nine changed the best price after a third edit. There were 630 newly legal second actions over the full panel, and six ordered prefixes where a dormant third beat every remaining original action. In 10,373 prefixes a best improving third had a designated parent disjoint from both previous parent regions.

**A minimal conflict occurs in `57-menu-near-1-42-8`.** Both single actions 7 and 8 score 631. Both orders still score 631 in box 42 with all eight priorities. After 7 then 8 only action 14 reaches 630. After 8 then 7 the best price remains 631, with actions 1, 2, 11, 12, 16 and stop tied. There is no common optimum. Stopping has minimax regret one. One membership test, presence of clade `9e0000000000000000000004000000000`, separates the two histories. Both have a 629 neighbor in a full TBR scan. The [four equal-price conflicts](A15-B15/d10-founder-conflicts.tsv) all belong to founder family 57. This is a concrete loss of information in a finite menu, with no independent generalization result.

Of 13,257 commuting pairs over all prices, the contrast `c00 − c01 − c10 + c11` was positive for 129 and negative for 38. The 16 nonzero neutral-pair contrasts were all adverse. No mixed pair beat its baseline and both singles. No three individually nonimproving active actions gave a strict gain. Screening all 48,133 triples with commuting pair faces found no nonzero third difference among their six order prices. For [six neutral bundles](A15-B15/d10-founder-bundles.tsv) with nonadditive pairs, replay all six orders independently, check the exact common endpoint and all requested joined clades, and verify 42 distinct intermediate and final topologies with Sankoff. The price screen alone does not prove common endpoints for the remaining triples.

[Local controls](A15-B15/d10-founder-menus.tsv) recovered 629 on 24/42 near and 12/42 far starts using greedily repriced steps. The exhaustive menu gave the same hit totals and a better endpoint price on three distant starts. A seeded-neutral first step gave 20/42 and 0/42. The exhaustive original 18 actions alone gave 23/42 and 12/42. These are retrospective subsets of a shared exhaustive scan. The full scan used 786,906 proposals, 230,917 illegal, 10,552,770 binary joins, 556,199 reference checks and 1,388 independent first-action endpoint verifications. No equal-time policy win is implied.

## Replay

From the checkout use the sibling results root with the archived A4, A13, A14, R21, ATG horizons and reversals campaigns. The archived reversals binary supplies the historical TBR donor interface. The standard-library Python harness is offline research code.

```bash
results=../ogi-phylo-results
tool=$results/larch3-A14-B14.nva7PCJK/replay/larch3
dest=$(mktemp -d)
bash tests/topology_family/a15_founders.sh "$tool" "$results" "$dest/run" "$dest/report"
for file in "$dest"/report/d10-founder*; do
  cmp "$file" "publication/A15-B15/${file##*/}"
done
```

The archive retains every initial clade set, construction edit, 590-row scan and selected action, all pair outcomes and third prices, changed splits and edge profiles, and a checked witness per legal first action. Action `-1` means stop. A dash in a continuation vector marks an illegal or already spent action. Keep lineages with the same numeric prefix together for future evaluation. This discovery track supplies no certificate pruning.
