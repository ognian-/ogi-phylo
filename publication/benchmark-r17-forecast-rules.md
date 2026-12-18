# Fixed scores and extension

For support i and price j, use maximum signed debit less price over its standalone inequality and all of its observed interaction rows. The last raw column supplies direct score D, clipped to [−8,1]. For spectral features, clip all columns to ±1, remove support averages and regress out a constant, width, debit, D, clipped D and log(1 + number of interaction rows). Reuse the R15 leading three surviving modes with ties. L is diagonal leverage divided by itself plus mean leverage. With no prices, D and L are zero.

Compute H = I(any observed payment while remembered) + ½ t/(1+t) + ½ k/(1+k), where t counts remembered snapshots with participation and k is the current number of interaction rows referencing this support. Only remembered records carry counters to the next decision. Crossing terms have no learned coefficients. Score in enumeration order on ties after rounding to 10⁻⁸.

Compare paid only, order, H, D, D+L/4, D+H/4 and D+(H+L)/4. Also test D+(H−L)/4, labeled stable. This last exploratory variation was added after the retrospective repeat staggered 32→48 smoke test and before scoring new R17 trials. A projected vector is charged at 80 bytes, with room for all 32 sites and four scalar fields.

Predeclare two margins for the retrospective direct-bonus ablation. The primary loss concerns all exclusions. A sensitivity case concerns only old support identities with a previous interaction, excluding otherwise unexposed identities. Keep all newly observed operands and every cut intact in both cases.
