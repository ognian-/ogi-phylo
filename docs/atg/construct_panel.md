# Fresh one-donor continuations after four jobs

The held panel uses synthetic seed 7719313. Its 64 distinct observation hashes are disjoint from all 1,728 earlier founders. This is a controlled comparison of alternative continuations on the same prefixes. These data have no bearing on the d1–d10 records.

## Design

The registration in `panel/plan.json` and the policy and spectral designs were pinned by `schedule/producer/start.json` before dispatch. The previous installed solver ran all 12 reference actions per founder, each with four two-job slices and an independent external replay. At the fourth job every trajectory had used four pure jobs. The full eight-job trajectories serve as a comparator. Their suffix prices play no role in the sampling rule or proposals.

We retained the actual fourth-job ordered witness and its shared grammar. Within each founder we grouped by rooted named shape in child-group order and kept the lexically first action in each group. This leaves 176 binary representatives across all 64 founders and one representative with a ternary node. Equal ordered shape need not imply interchangeable grammar. Outcomes are attributed only to the 177 selected checkpoints. All 768 actions remain in the reference comparison.

A retrospective check found 758 distinct checkpoint source files across these groups. All 100 repeated shapes had multiple source hashes. None varied in eight-job score or between available reference proof floors. Different file hashes can also reflect serialization order. This agreement supports testing shape compression for the near horizon. It says little about later grammar recombination.

For each binary checkpoint, the ordered policy keeps the first best eligible move and its best reply. Lookahead evaluates the best reply to every tied best first move. Wide considers every strictly improving nearest-neighbor interchange at both stages. A proposal can stop earlier. The two stalled branches in each restricted arm were retained. No wide branch stalled.

The native solver generated a concrete tree or an explicit skip for each of the 531 arms. After the spectral forecast lock, the solver independently restored each checkpoint, constructed the requested proposal once, reoptimized the shared grammar and attempted a global proof. We checked equality of the proposal fields and donor bytes, the original checkpoint bytes, named leaf observations, fixed reference and actual mutation cost. Each solve used 500 million construction work units, 12 million proof units and 120 million verification units as ceilings. No additional search rounds ran. A separate process replayed each branch. The unmodified ternary restore received the same proof ceiling.

## Checked results

Each total sums the lowest checked score for each of the 64 founders. The registered primary comparison was lookahead versus ordered on binary representatives. Its saving of nine comes from just four founders. The secondary wide comparison is the stronger lead. Intervals are percentile intervals from 5,000 paired whole-founder resamples with seed 7719313, including ties.

| Binary arm | Total | Saving over ordered | 95% interval | Founders better / tied / worse |
|---|---:|---:|---:|---:|
| Ordered | 20,784 | 0 | – | 0 / 64 / 0 |
| Lookahead | 20,775 | 9 | 1–22 | 4 / 60 / 0 |
| Wide | 20,577 | 207 | 161–256 | 51 / 13 / 0 |

The full reference menu went from 21,283 at job four to 20,776 at job eight. Compared with that endpoint, wide won on 50 founders, tied 13 and lost one. The loss came from the founder with the ternary branch. Keeping the better of wide and the original menu reduced the total by 205 to **20,571**. This combined score requires both menus. It is an opportunity estimate with extra work.

All 531 paid-policy branches passed independent replay, including four explicit skips. **No immediate chart beat its proposed price.** This makes the extra chart gain a constant target here. To discriminate among continuation forecasts, test later trajectories or pay for complementary donors.

All branches supplied verified global endpoints. Each binary arm summed to 14,793 when retaining the largest verified lower endpoint per founder. Lookahead tied ordered on every founder. Wide raised `test-004` from 209 to 210 and lowered `test-016` from 242 to 241. Keeping the strongest checked endpoint across these arms and references yields 14,794. The reference schedule used a much smaller proof budget and had no floor on three founders. Changes from that schedule cannot isolate a contribution from construction.

| Binary arm, 176 restarts | Construction work | All native work | Solve CPU seconds | External replay CPU seconds |
|---|---:|---:|---:|---:|
| Ordered | 15,448,662 | 2,502,355,114 | 79.51 | 223.73 |
| Lookahead | 15,449,172 | 2,502,403,724 | 79.26 | 224.10 |
| Wide | 16,567,487 | 2,505,568,302 | 78.50 | 217.73 |

Wide used 7.2% more construction work and 0.13% more native work than ordered. Peak metered construction storage across all arms was 522,696 bytes. The native work sum includes the restart, grammar, construction, proof and internal verification counters. The standalone probes for the lock used another 36.36 CPU seconds. The common reference runs used 696.69 solver and 808.91 external replay CPU seconds. Each binary policy occupied a fixed CPU lane on a shared host. Timing differences should be remeasured before drawing a speed conclusion.

## How wide finds savings

Among 176 ordered binary shapes, 40 had multiple best first moves. Lookahead improved the literal in 14 cases for a total of 51. Wide improved 142 literals relative to ordered for a total of 676. These are counts over diagnostic branches. The registered comparison uses one minimum per founder.

Of the 140 branches where wide outperformed lookahead, 51 used a cheaper first step, 46 an equally priced step and 43 a costlier step. In the last group the initial choice still strictly improved the input tree. Its larger second gain more than repaid the difference, saving 162 in aggregate. Comparing only the best first-step ties would miss this mechanism.

The ordered proposal matched the sixth-job reference score on all 176 representatives and the eighth-job reference on 175. For `test-005/cross` the restricted menu stalled at 474, while the reference used repair and later reached 468. Consequently ordered is a close control, with one observed exception.

## Ternary control

The only fresh ternary occurred at `test-026/cross`. Ordinary uses the first binary refinement with one eligible move. Resolve considers all three refinements. Direct uses the native exchange. At a single admission these all reached 178 with checked global floor 134. Restoring the unmodified checkpoint gave 183 with the same floor. The original continuing trajectory reached 178 at job six and 174 at job eight. One example gives no basis to choose among these methods.

## Recheck the archive

Run in `docs/atg` with the research Python environment and an intact sibling results directory. The old installation, helper and source pins must still match. The commands below reconstruct the recorded tables from the saved inputs and replay receipts. They do not rerun timed commands.

```sh
Q="$HOME/github/ogi-phylo-results/atg-construct.Ds7nvgQZ"
I="$Q/final/install"
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
python -B construct_panel_test.py
python -B construct_panel.py "$Q" --cpus 0,1,2 --check
python -B construct_panel_snapshots.py "$Q" --check
python -B construct_panel_donors.py "$Q" --install "$I" --cpus 0,1,2 --check
python -B construct_spectral.py "$Q" --check
python -B construct_panel_admit.py "$Q" --install "$I" --cpus 0,1,2 --check
python -B construct_panel_control.py "$Q" --install "$I" --cpu 0 --check
python -B construct_panel_grade.py "$Q" --check
```

For a new archive, first generate the fixed-seed inputs with `construct_panel_fresh.py ARCHIVE --workers 3` next to the named historical directories. Store the policy freeze and spectral plan before running the producer. Run the above phases without `--check` in order. Separate pilot directories under `panel` used earlier founders only and do not enter any held estimate. Repeating this seed tests reproducibility. It does not create an independent holdout.
