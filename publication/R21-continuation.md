# R21 · Continuing d10 with a smaller bank

A 64-pass continuation of the R20 development checkpoint cost **38.364
billion work units** with a compact starting bank. The R20 development
run spent 133.821 billion. The new fractional fit rose to 624.28725292.
The [independent replay](../../ogi-phylo-results/larch3-r21.e5SIe8JE/variants/native-c64/verified.json)
still certified **625** against a 629 tree including UA 0. None of these
warm starts qualifies as a [launch from the founder](R21-gate.md).

## What cost the most?

At pass 472 the full bank contained 210,016 rows. Another three passes
cost 31.846 billion units. The active LP refits took only 0.267 billion.
Parity separation spent 14.852 billion tracking which original rows
contributed to each eliminated row. Modular cut proposals cost 4.219
billion and restoring the bank cost 3.806 billion. The
[metered calls](../../ogi-phylo-results/larch3-r21.e5SIe8JE/variants/ledger.tsv)
can nest. The producer's total counts each charge once.

The [parity separator](../src/topology_certify_round.cpp) now uses one
bit per installed pivot plus one temporary bit for the row under
consideration when this reduces storage during wide edits. A row that
fails to install a pivot cannot participate in a later reduction. The
separator expands each priced combination in increasing original row
order to preserve the order of addition and the cut recipe.

| Full bank | Passes | Parity before, billions | Parity after, billions | Total before, billions | Total after, billions |
|---|---:|---:|---:|---:|---:|
| Public 224 | 4 | 1.367 | 0.050 | 15.240 | 13.924 |
| Development 224 | 4 | 1.335 | 0.051 | 14.909 | 13.625 |
| Public 472 | 3 | 14.852 | 0.098 | 31.846 | 17.092 |

Each pair produced byte-identical trees, proofs and discovery files.
The public comparisons used the original prototype. The development
comparison used the guarded implementation. The
[regression](../tests/topology_certify/production_widen.cpp) covers a
65-edge odd cycle and a second cycle that reuses the temporary slot.
It checks the two exact cuts and rollback on a work limit.

A separate experiment stored modular residues in an indexed array.
Together with the parity change it reduced the public totals to 11.891
and 14.814 billion with identical outputs. That experiment remains
private. Its potential saving was smaller after trimming the bank.

## What must a checkpoint keep?

The [snapshot writer](../src/topology_certify_discovery_state.cpp)
can retain the active set, positive payments and named basis rows,
including zero-mass rows. It follows each cut to its primitive inputs
and each paired or triple projection to its earlier operands. It preserves
relative order and translates all surviving row references. The writer
rechecks the exact packing and computes the matrix digest directly from
the selected rows. Loading reconstructs every retained inequality and
checks the digest and packing again.

The [controller](../src/topology_certify_wide.cpp) tries this only at
the end of a completed wide-edit stage with a nonempty mask and payment
slate. Intermediate snapshots retain the full bank. An outstanding branch
log requires the original row numbers, so it also retains the full bank.
A failed save leaves the previous complete snapshot in place. The
[round-trip test](../tests/topology_certify/discovery_state.cpp) covers
rebased virtual operands, cut inputs, basic rows, interruption and
invalid payments or masks.

From public pass 224, four passes with the native save path reproduced
the full fit of 623.41400203 and its proof. The final checkpoint shrank
from 134,469 rows to 512 and from 44,742,261 bytes to 192,176 bytes.
Both saved 175 basis keys. The
[next full restore](../../ogi-phylo-results/larch3-r21.e5SIe8JE/variants/native-aa/result.json)
cost 15,679,890 units and opened at exactly 623.41400203. Four further
passes reached 623.43063272 at a total cost of 4.480 billion units.

## Longer continuations

The following comparisons start at pass 224 and finish at pass 288.
Both compact starts came from a diagnostic conversion of the R20 bank
after full validation. Conversion rebuilt the selected rows, checked
the old packing and wrote a new checkpoint. The converted inputs had
504 and 445 rows respectively. The table counts continuation work
including restore. It excludes offline preparation, which required
reading the full bank first. The native save above avoids that extra
read. The compact public path included guarded parity. The compact
development path also included the new final save and
[probe schedule](R21-paths.md).

| Path | Fit | Verified lower | Work, billions |
|---|---:|---:|---:|
| [Public full](R20-public-cold-stages.tsv), stage 13 | 623.45273618 | 624 | 95.051 |
| [Public compact](../../ogi-phylo-results/larch3-r21.e5SIe8JE/variants/tiny-a64/result.json) | 623.47115170 | 624 | 27.145 |
| [Development full](R20-d10-stages.tsv), pivot-public2 | 624.19882936 | 625 | 133.821 |
| [Development compact](../../ogi-phylo-results/larch3-r21.e5SIe8JE/variants/native-c64/result.json) | 624.28725292 | 625 | 38.364 |

Removing dormant rows can change later prices in either direction.
In four-pass controls with unchanged R20 search code the smaller bank
gained 0.00691 on the public path and lost 0.00231 on the development
path. Keeping the last 2,048 primitives and 256 cuts also gave mixed
results after 16 passes. The proof-only public control opened at
623.03132324, well below the checkpoint's 623.40523836.

The [archive notes](../../ogi-phylo-results/larch3-r21.e5SIe8JE/variants/README.md)
explain the builds, controls and ledger regeneration. Each completed
trial used the installed R20 checker on a fresh directory containing
only the output tree and proof.
