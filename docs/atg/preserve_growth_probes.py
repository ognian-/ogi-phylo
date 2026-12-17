"""Generate challenging but fractional prices at opposite sides of site splits."""

from time import monotonic

import active_parity as ap
import numpy as np
from active_parity import model, restore
from preserve_growth import load


def explore(a):
    s = load(a)
    h = model(s.bank)
    chosen = s.act[s.y > 1.0e-9]
    ap.add(h, s.A[chosen], s.B[chosen])
    t = monotonic()
    _, x, y, chosen = restore(s.bank, s.A, s.B, chosen, h)
    old = s.x[: s.bank.sites]
    interesting = np.argsort(np.abs((old % 1) - 0.5), kind="stable")
    pts = []
    axes = []
    paid = []
    for j in interesting[: a.sites]:
        if abs(old[j] - round(old[j])) < 1.0e-6:
            continue
        for direction in (0, 1):
            bound = int(np.floor(old[j]))
            lo, hi = (bound + 1, np.inf) if direction else (0, bound)
            h.changeColBounds(j, lo, hi)
            v, x, y, chosen = restore(s.bank, s.A, s.B, chosen, h)
            h.changeColBounds(j, 0, np.inf)
            print(
                "probe",
                int(j),
                direction,
                round(v, 8),
                round(monotonic() - t, 2),
                flush=True,
            )
            if v <= 624.000001:
                pts.append(x)
                axes.append((int(j), bound, direction))
                paid.extend(
                    (len(pts) - 1, i, z)
                    for i, z in zip(chosen, y, strict=True)
                    if z > 1.0e-9 and i in s.keys
                )
        if len(pts):
            np.savez(
                s.q / f"{a.name}.npz",
                points=np.array(pts),
                axes=np.array(axes),
                paid=np.array(paid),
                size=len(s.B),
            )
    print("ready", len(pts), len(chosen), flush=True)


if __name__ == "__main__":
    cli = ap.args(__doc__)
    cli.add_argument("source")
    cli.add_argument("name")
    cli.add_argument("--sites", type=int, default=10)
    explore(cli.parse_args())
