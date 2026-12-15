# E3. Measuring sibling choices across three prefixes

[Readouts](flow_hull.py) · [Dense checks](flow_hull_test.py) · [Single-prefix construction](geo_hull.md) · [Design](geometry_design.md)

For each of three observed inputs, apply all eleven present-day offers separately to that earlier input. Hold fixes the comparison. These are retrospective measurements available at the final decision. The calculation reads no search outcome. It keeps both named roots separate through scoring and then averages their summaries equally.

## Where the view enters

Within a root, a stored parent genome gives one Cartesian product over eight binary sibling slots. The physical menu is the union of those products. The relaxed menu pools choices slot by slot. A donor package can add several physical labels. Count each newly attainable eight-bit tuple once.

For slot i, choice v and action a, take the fraction of the action's newly attainable tuples at this root which choose v at i. Set it to zero if there is no new tuple. The weighted sum of the eleven action vectors gives a slot fingerprint. Normalize it to unit length, leaving zero unchanged. Append that fingerprint to the slot's own one-hot coordinate. The eight view sets containing physical features each define one placement.

Let F contain the eight differences of the two fingerprints in each slot. For two tuples with bit difference d, squared distance in this placement is

$$
2\lVert d\rVert^2 + \lVert dF\rVert^2.
$$

Fingerprints live in a common space. Cross-slot terms therefore survive. The implementation uses the positive semidefinite square root of the action Gram matrix to give all view selections the same eleven-dimensional coordinate convention. Rotating the input feature columns leaves this representation unchanged.

## Probes and limitations

Eight fixed Gaussian directions (seed 814108) are shared across offers, roots, times and placements. The isotropic readout compares the full placement with the same one-hot probes. For conditional probes the center is the negative per-slot parsimony message to a common parent state word. Draw the words at eight equally spaced mid-quantiles of the ordered distinct reference, stored and optimal prefix words, including winners under both physical and relaxed menus. A small bank can repeat words under different tilts. Compare each tilted query with its unperturbed center. Only the center carries the original conditional cost interpretation.

For each query, compute the best physical tuple, support gain over hold and deficit to the relaxed menu. Report mean, win fraction, peak, deficit, deficit reduction, fraction winning where hold had a deficit, gain change versus the reference probe and standard deviation. The margin readout reports ordinary score gap, radius in the enlarged placement, ties, isolation, one-hot radius, radius loss, winner change versus the reference probe and fraction with alternatives within unit radius. Each radius minimizes slack divided by distance over all other physical tuples. Ties give zero. Empty competitor sets have zero numeric margins and their own indicator. These describe stability within a fixed root. They cannot certify future parsimony gains or safety against root switching.

The [common driver](flow_grid.py) fits the current and lagged summaries separately. Two direction laws, two summaries, two clocks and eight placements give 64 planned rows. The eight probes per menu are a finite common sample. No exact Gaussian width or held-out advantage follows from these calculations.

Run the fixture checks with NumPy 2 and the project test dependencies.

~~~sh
OPENBLAS_NUM_THREADS=1 python3 -B docs/atg/flow_hull_test.py -v
~~~

These tests enumerate legal tuples directly from physical keys, compare support and exact radii against explicit enlarged coordinates, change future inputs and verify invariance under orthogonal feature rotations. They also cover zero and invalid features.
